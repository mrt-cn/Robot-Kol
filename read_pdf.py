import PyPDF2
import sys

def read_pdf(file_path, output_path):
    try:
        with open(file_path, 'rb') as file:
            reader = PyPDF2.PdfReader(file)
            text = ""
            for page in reader.pages:
                text += page.extract_text() + "\n"
            with open(output_path, 'w', encoding='utf-8') as out_file:
                out_file.write(text)
    except Exception as e:
        print(f"Error: {e}")

if __name__ == "__main__":
    if len(sys.argv) > 2:
        read_pdf(sys.argv[1], sys.argv[2])
    else:
        print("Please provide a PDF file path and an output file path.")
